# Disco Flight Assistant — Debugging Plan
## Three Confirmed Bugs: DCS-BIOS Data Flood, Aircraft Detection Failure, TTS Light Inert

**Version:** 1.0  
**Generated for:** Agentic AI coding assistant  
**Prerequisite:** DCS World is running with an F-4E Phantom II loaded into a mission. Disco Flight Assistant is running. UDP port 7778 is confirmed active (green light on Connection tab).

---

## Overview of Symptoms and Root Cause Hypotheses

Before executing any steps, the AI must understand what the observed symptoms indicate at the protocol level.

### Symptom 1 — DCS-BIOS Code textbox flooding with raw data lines

**Observed format of each line:**
```
[HH:MM:SS]  <hex_number>  <4b|2b>  <number 19-36>  dropped
```

**What this means:**  
DCS-BIOS communicates by broadcasting a binary UDP export stream on port 7778. This stream encodes the state of every cockpit control as a sequence of frames. Each frame contains:
- A sync word (`0x55 0x55 0x55 0x55`)
- An address (2 bytes)
- A count/length byte
- Data bytes

The pattern `<hex> <4b|2b> <number> dropped` is not a Disco command confirmation. It is **raw DCS-BIOS export frame data being misrouted into the DCS-BIOS Code debug display**. The word "dropped" and the byte-count codes (`4b` = 4 bytes, `2b` = 2 bytes) confirm the application is intercepting the inbound DCS-BIOS export stream — the data DCS sends *out* to external tools — and feeding it to the debug output as if it were outbound command data.

**Root cause hypothesis:** The UDP socket listener for the DCS-BIOS export stream (read path) is wired — correctly or incorrectly — to `DiscoDebugPanel::AppendDCSBIOS()`. Only outbound *commands sent to DCS-BIOS* (write path) should feed that function. The inbound export stream should feed a separate parser.

---

### Symptom 2 — Aircraft Module shows "None Detected"

**What this means:**  
DCS-BIOS exports an `AircraftName` address in its export stream that contains the string identifier of the currently loaded aircraft (e.g., `"F-4E"` or `"F-14B"`). If this field is "None Detected," one of the following is true:
- The export stream parser is not running or is discarding frames before reaching the `AircraftName` address.
- The `AircraftName` address offset being used in code does not match the actual DCS-BIOS address for the current module version.
- The parser is receiving data but the string extraction logic contains a bug (null termination, encoding, offset math).
- The correct UDP data is arriving but the result is never written to the Connection panel UI.

---

### Symptom 3 — TTS light remains red

**What this means:**  
`DiscoDebugPanel::SetTTSActive(true)` is never being called when TTS generates output, or TTS is not generating output at all. This is a separate issue from DCS-BIOS and must be diagnosed independently. Two possible root causes:
- TTS subsystem is not producing audio (configuration, device, or engine error) — so there is genuinely nothing to signal.
- TTS is producing audio but the signal path to `SetTTSActive()` is broken or not implemented.

---

## Debugging Sequence

Work through the three bug tracks in this order. Bug 1 must be resolved before Bug 2 can be verified, because the flooding obscures the export stream parser's behavior.

---

## Bug Track 1 — DCS-BIOS Data Flood in Debug Textbox

### Goal
Stop raw DCS-BIOS export frames from appearing in the DCS-BIOS Code textbox. Ensure only outbound command strings written *by Disco to DCS-BIOS* appear there.

---

### Step 1.1 — Locate the UDP socket implementation

Search the codebase for the UDP receive loop. Look for:
- `recvfrom`, `recv`, `WSARecvFrom`, or equivalent socket receive calls
- Classes or files named with patterns like: `DCSBIOSConnection`, `UDPListener`, `DCSBIOSReceiver`, `ExportParser`, `SocketReader`
- Any `std::thread` or `wxThread` subclass that runs a loop reading from a UDP socket

**Expected finding:** One class or function that reads raw bytes from the UDP socket bound to port 7778.

**Action:** Record the exact file and function name where received UDP bytes are handled. This is the **inbound path**.

---

### Step 1.2 — Locate the DCS-BIOS command send implementation

Search for the outbound write path. Look for:
- `sendto`, `send`, `WSASendTo`, or equivalent
- Functions named like: `SendCommand`, `WriteToDCS`, `DCSBIOSSend`, `SendDCSBIOSCommand`
- Any code that formats a string like `"UFC_MASTER_ARM 1\n"` and sends it via UDP to DCS-BIOS (destination port is typically 7778 or a configured command port)

**Expected finding:** One function or method that formats a command string and sends it to DCS-BIOS.

**Action:** Record the exact file and function name. This is the **outbound path**.

---

### Step 1.3 — Trace what calls AppendDCSBIOS()

Search the entire codebase for every call to `AppendDCSBIOS()` or every post of `EVT_DEBUG_DCSBIOS_SENT`.

**Expected finding (correct):** Only the outbound send path from Step 1.2 should call `AppendDCSBIOS()`.

**Actual finding (buggy):** The inbound receive path from Step 1.1 is also calling `AppendDCSBIOS()`, or it is posting `EVT_DEBUG_DCSBIOS_SENT` with raw frame bytes.

---

### Step 1.4 — Understand the DCS-BIOS export frame format

Before fixing, the AI must understand what the inbound data is. DCS-BIOS export frames follow this binary structure:

```
Sync:    0x55 0x55 0x55 0x55   (4 bytes — marks start of a new data block)
Address: 2 bytes little-endian  (cockpit control address)
Count:   2 bytes little-endian  (number of data bytes following)
Data:    Count bytes            (the value at this address)
```

The "dropped" text and `4b`/`2b` codes in the observed debug output are consistent with a logging statement that was placed inside the frame parser and left in, formatted as:

```
[timestamp]  0x<address_hex>  <count>b  <some_counter>  dropped
```

The word "dropped" suggests a frame was received but not matched to a known address — a normal occurrence for addresses the application has not registered interest in.

**Action:** Search for the string literal `"dropped"` in all source files. Find the log or output call that generates this line.

---

### Step 1.5 — Identify and isolate the "dropped" log statement

After finding the `"dropped"` string:

1. Examine which function contains it.
2. Determine if this function is calling `AppendDCSBIOS()` or posting `EVT_DEBUG_DCSBIOS_SENT`.
3. If it is — this is the bug. This logging statement was intended as an internal diagnostic trace and was incorrectly routed to the UI debug output.

**Fix:** Remove the call to `AppendDCSBIOS()` (or the event post) from the frame drop logger. Replace it with a silent internal log (e.g., `wxLogDebug()`) or remove it entirely. The DCS-BIOS Code textbox must only receive output from the **outbound command sender**.

---

### Step 1.6 — Verify the inbound/outbound path separation

After the fix:

1. Confirm the inbound UDP receive function does **not** call `AppendDCSBIOS()` anywhere in its call chain.
2. Confirm the outbound command send function **does** call `AppendDCSBIOS()` (or posts `EVT_DEBUG_DCSBIOS_SENT`) immediately after successfully sending data.
3. If the outbound send function does not currently call `AppendDCSBIOS()`, add the call now:

```cpp
// In the outbound DCS-BIOS command send function, after sendto() succeeds:
wxCommandEvent* evt = new wxCommandEvent(EVT_DEBUG_DCSBIOS_SENT);
evt->SetString(wxString::FromUTF8(commandString));
wxQueueEvent(debugPanelPtr, evt);
```

---

### Step 1.7 — Test Step 1 fix

With DCS running the F-4E mission:

1. Switch to the Debug tab.
2. Select `Direct Pilot Control` from the Mode dropdown.
3. The DCS-BIOS Code textbox should now be **empty and silent** — no flooding.
4. Speak a direct control command (e.g., *"master arm on"*).
5. The Received textbox should show the transcribed text.
6. The DCS-BIOS Code textbox should show **one line** with the command sent (e.g., `UFC_MASTER_ARM 1`).
7. If the textbox remains empty after speaking a valid command, the outbound signal path from Step 1.6 is missing — add it.

**Pass criteria:** No flooding. One line per command spoken.

---

## Bug Track 2 — Aircraft Module Shows "None Detected"

### Goal
Correctly identify and display the active aircraft module from the DCS-BIOS export stream.

**Prerequisite:** Bug Track 1 must be in progress or resolved so that the inbound export stream parser is known to be receiving data (the green connection light confirms UDP data is arriving).

---

### Step 2.1 — Confirm the export stream parser is running

Search for the class or thread responsible for parsing the inbound DCS-BIOS export stream. It should:
- Maintain a state machine that reassembles frames from the raw byte stream
- For each completed frame, look up the address against a registered address map
- Call registered callbacks or update state when a known address is received

**If no such parser exists:** The application has a critical architectural gap. A frame parser must be implemented (see Step 2.7 for a reference implementation outline). Skip to Step 2.7.

**If a parser exists:** Continue to Step 2.2.

---

### Step 2.2 — Find the AircraftName address registration

DCS-BIOS assigns a fixed address to `AircraftName` (also sometimes called `DCS_BIOS_VERSION` or found in the common addresses block). The address for `AircraftName` in DCS-BIOS is:

```
Address: 0x0000
Length:  16 bytes (null-terminated ASCII string)
```

Search the codebase for:
- The hex value `0x0000` used as an address lookup key
- String literals `"AircraftName"`, `"aircraft_name"`, `"AIRCRAFT_NAME"`
- Any address constant defined as `0` or `0x0000` in a DCS-BIOS address map

**Expected finding:** A registration like:
```cpp
parser.RegisterAddress(0x0000, 16, &OnAircraftNameReceived);
```

**If not found:** The `AircraftName` address is not registered with the parser. This is the bug. Proceed to Step 2.5.

**If found:** Continue to Step 2.3.

---

### Step 2.3 — Trace the AircraftName callback to the UI

Find the callback or handler that fires when address `0x0000` data is received. Trace the call chain from that callback to the UI update on the Connection panel (`DiscoConnectionPanel`).

The chain should be:
```
Parser receives address 0x0000 data
  -> OnAircraftNameReceived(bytes) called
    -> Extract null-terminated string from bytes
      -> Post event or call method on DiscoConnectionPanel
        -> DiscoConnectionPanel::SetAircraftName(name) called
          -> m_aircraftLabel->SetLabel(name)
          -> m_aircraftLabel->Refresh()
```

**Check each link in this chain.** Find where it breaks.

---

### Step 2.4 — Common string extraction bugs to check

If the callback exists but `SetAircraftName()` receives an empty or garbage string, check the following:

**Bug A — Incorrect string length or null termination:**
```cpp
// WRONG — may read past null terminator or stop too early
std::string name(reinterpret_cast<char*>(data), length);

// CORRECT — stop at first null byte
std::string name(reinterpret_cast<char*>(data));
// or
std::string name(reinterpret_cast<char*>(data), strnlen(reinterpret_cast<char*>(data), length));
```

**Bug B — Off-by-one in address matching:**
The DCS-BIOS frame parser may compare received address to `0x0000` using an incorrect comparison (e.g., comparing only the low byte). Verify the address comparison uses the full 16-bit address value.

**Bug C — Endianness:**
DCS-BIOS addresses are little-endian 16-bit values. If the parser reads `address = (buf[0] << 8) | buf[1]` instead of `address = buf[0] | (buf[1] << 8)`, address `0x0000` will still be `0x0000` (since both bytes are zero), but other addresses will be wrong. Test by also checking if any other address-dependent feature works.

**Bug D — UI update not on main thread:**
If `SetAircraftName()` is called from the parser thread directly (not via `wxQueueEvent`), the label update may silently fail or crash. Verify the UI update is marshalled to the main thread:

```cpp
// In parser callback (background thread):
wxCommandEvent* evt = new wxCommandEvent(EVT_AIRCRAFT_NAME_UPDATED);
evt->SetString(wxString::FromUTF8(aircraftName));
wxQueueEvent(connectionPanelPtr, evt);
```

**Fix whichever bug is found and continue to Step 2.6.**

---

### Step 2.5 — Implement AircraftName address registration (if missing)

If the `AircraftName` address is not registered with the parser, add it now.

**The DCS-BIOS common.json defines AircraftName as:**
- Address: `0x0000`
- Type: string
- Max length: 16 bytes

**Add registration in the parser initialization code:**

```cpp
// Register interest in AircraftName at address 0x0000, 16 bytes
parser.RegisterStringAddress(0x0000, 16, [this](const std::string& name) {
    // name is the null-terminated aircraft identifier string from DCS-BIOS
    // e.g., "F-4E" when the F-4E Phantom II is loaded
    wxCommandEvent* evt = new wxCommandEvent(EVT_AIRCRAFT_NAME_UPDATED);
    evt->SetString(wxString::FromUTF8(name.c_str()));
    wxQueueEvent(connectionPanelPtr, evt);
});
```

In `DiscoConnectionPanel`, bind the event and update the label:

```cpp
Bind(EVT_AIRCRAFT_NAME_UPDATED, [this](wxCommandEvent& e) {
    wxString name = e.GetString();
    if (name.IsEmpty() || name == wxT("\0")) {
        m_aircraftLabel->SetLabel(wxT("None Detected"));
    } else {
        m_aircraftLabel->SetLabel(name);
    }
    m_aircraftLabel->Refresh();
    Layout();
});
```

---

### Step 2.6 — Verify DCS-BIOS frame sync is working

If registration exists and the callback fires but with garbage data, the frame sync state machine may be misaligned. The DCS-BIOS export protocol requires detecting the sync word `0x55 0x55 0x55 0x55` to align the frame boundary. If sync detection is broken, all address values will be offset and no addresses will match.

**Check the sync detection logic.** A correct implementation:

```cpp
// Sync state machine — must see four consecutive 0x55 bytes
enum SyncState { WAIT_FOR_SYNC_1, WAIT_FOR_SYNC_2, WAIT_FOR_SYNC_3, WAIT_FOR_SYNC_4, IN_FRAME };

// On each received byte:
switch (state) {
    case WAIT_FOR_SYNC_1: if (b == 0x55) state = WAIT_FOR_SYNC_2; break;
    case WAIT_FOR_SYNC_2: if (b == 0x55) state = WAIT_FOR_SYNC_3; else state = WAIT_FOR_SYNC_1; break;
    case WAIT_FOR_SYNC_3: if (b == 0x55) state = WAIT_FOR_SYNC_4; else state = WAIT_FOR_SYNC_1; break;
    case WAIT_FOR_SYNC_4: if (b == 0x55) state = IN_FRAME;         else state = WAIT_FOR_SYNC_1; break;
    case IN_FRAME:        // read address (2 bytes), count (2 bytes), then count data bytes
        break;
}
```

**If sync detection is absent or incorrect:** Fix it using the above pattern before proceeding.

---

### Step 2.7 — Reference frame parser implementation outline (if parser is absent)

If no DCS-BIOS export parser exists, implement the following minimal parser. This is an outline for the coding AI — implement it as a class with its own thread.

```
Class: DCSBIOSExportParser
Thread: Background thread reading from UDP socket on port 7778

State machine per byte received:
  State 0 (SYNC): Accumulate 0x55 bytes. When 4 consecutive 0x55 seen -> State 1
  State 1 (ADDR_LO): Store byte as low byte of address -> State 2
  State 2 (ADDR_HI): Store byte as high byte of address. address = (hi << 8) | lo -> State 3
  State 3 (COUNT_LO): Store byte as low byte of count -> State 4
  State 4 (COUNT_HI): Store byte as high byte of count. count = (hi << 8) | lo -> State 5
  State 5 (DATA): Accumulate 'count' data bytes into a buffer.
                  When 'count' bytes collected:
                    Look up 'address' in registered address map.
                    If found: call registered callback with data buffer.
                    If not found: discard (this is the "dropped" case from Bug 1).
                    -> Return to State 1 (not State 0 — sync is maintained within a packet)
                    Special case: if address == 0x5555, a new sync word has begun -> State 1

Registration API:
  RegisterAddress(uint16_t address, uint16_t length, Callback cb)
  RegisterStringAddress(uint16_t address, uint16_t maxLength, StringCallback cb)

On UDP receive:
  Pass each received byte individually through the state machine.
  DCS-BIOS sends UDP datagrams; each datagram may contain multiple frames.
  Process all bytes in each datagram before waiting for the next.
```

---

### Step 2.8 — Test Step 2 fix

With DCS running the F-4E mission:

1. Switch to the Connection tab.
2. Within 2–3 seconds of Disco starting (or immediately if already running), the `Active Aircraft Module` label should update from `None Detected` to `F-4E` (or the exact string DCS-BIOS exports for the F-4E Phantom II module).
3. If it shows a different string (e.g., a partial name or garbled text), recheck Step 2.4 Bug A (null termination).
4. If it still shows `None Detected` after 10 seconds with DCS running the mission, add a temporary `wxLogDebug()` call inside the address `0x0000` callback to confirm it is being called at all.

**Pass criteria:** Connection tab shows `F-4E` (or the correct aircraft string) within a few seconds of Disco connecting.

---

## Bug Track 3 — TTS Light Remains Red

### Goal
Ensure the TTS status light turns green when TTS is generating audio output, and returns to red when audio ends.

**Note:** This bug is independent of DCS-BIOS. Diagnose it even if Bug Tracks 1 and 2 are not yet resolved.

---

### Step 3.1 — Determine if TTS is producing any audio at all

Before investigating the signal path, confirm whether the TTS engine is generating audio.

**Test:** Switch to the Debug tab. Select `Banter Mode`. Speak any phrase. Watch the Received textbox.

- **If Received textbox shows the transcribed text:** ASR is working. The application received your speech. Now determine if TTS is being triggered.
- **If Received textbox shows nothing:** ASR is not working. Stop and resolve ASR before continuing with TTS debugging.

**Test:** With a valid mode selected, speak a phrase that should trigger banter (e.g., *"that was close"* or any phrase while in Educational mode). Listen for audio from the speakers.

- **If you hear TTS audio from the speakers:** TTS is working, but the signal to `SetTTSActive()` is broken. Go to Step 3.3.
- **If you hear no audio:** TTS is either not being triggered or the audio output device is wrong. Go to Step 3.2.

---

### Step 3.2 — Diagnose TTS audio output failure

**Step 3.2a — Check TTS engine initialization:**

Search for the TTS engine initialization code. Look for:
- Windows SAPI: `CoCreateInstance`, `ISpVoice`, `SpFindBestToken`
- Third-party TTS: library init calls, API key setup, engine constructors

Add a temporary log statement after TTS init that writes to `wxLogDebug()` or a file:
```cpp
wxLogDebug("TTS engine initialized: %s", ttsEngine.IsReady() ? "YES" : "NO");
```
Run the application and check the debug log.

**Step 3.2b — Check audio output device:**

Go to the Sound tab. Verify the Output Device dropdown shows the correct speaker or headset. If it shows the wrong device, select the correct one. If no devices are listed, the audio device enumeration is broken — fix device enumeration before proceeding.

**Step 3.2c — Check if TTS Speak() is being called:**

Find the function that calls the TTS engine's speak/synthesize method. Add a temporary log before the call:
```cpp
wxLogDebug("TTS Speak() called with text: %s", textToSpeak);
ttsEngine.Speak(textToSpeak);
```
If this log never appears after speaking in banter or educational mode, the call chain from voice command processing to TTS is broken. Trace back from the TTS speak call to find where the chain is severed.

**Step 3.2d — Verify banter mode content exists:**

If banter mode is selected and speech is recognized but TTS is never called, check whether the banter response pool is populated. An empty banter pool would result in no TTS call. Add a temporary log:
```cpp
wxLogDebug("Banter pool size: %zu", banterPool.size());
```

---

### Step 3.3 — Trace the SetTTSActive() signal path

If TTS audio is confirmed working (you can hear it) but the light stays red, the signal path is broken.

**Step 3.3a — Find where TTS audio playback begins and ends:**

Search for the TTS speak call and any completion callback. In Windows SAPI this is typically:
- Start: immediately before or after `ISpVoice::Speak()` is called
- End: a `WaitForNotifyEvent` loop, a `SPEI_END_INPUT_STREAM` event, or a completion callback

In other TTS systems, look for:
- An `OnTTSStarted()` / `OnTTSFinished()` callback pair
- A thread that blocks on TTS playback then returns

**Step 3.3b — Confirm SetTTSActive() calls exist at these points:**

Immediately before (or when) TTS playback begins:
```cpp
wxQueueEvent(debugPanelPtr, []{ /* SetTTSActive(true) */ });
// OR directly if on main thread:
debugPanel->SetTTSActive(true);
```

Immediately after TTS playback ends:
```cpp
wxQueueEvent(debugPanelPtr, []{ /* SetTTSActive(false) */ });
```

**If these calls are absent:** Add them now. Use `wxQueueEvent` with `EVT_DEBUG_TTS_STATE` (defined in the Debug tab spec) if TTS runs on a background thread.

**Step 3.3c — Confirm debugPanelPtr is valid:**

If the pointer to `DiscoDebugPanel` used in the TTS callback is null or stale, the event will be silently dropped or crash. Add a null check:
```cpp
if (debugPanelPtr != nullptr) {
    auto* evt = new wxCommandEvent(EVT_DEBUG_TTS_STATE);
    evt->SetInt(1);  // 1 = active
    wxQueueEvent(debugPanelPtr, evt);
}
```

Verify `debugPanelPtr` is set when `DiscoDebugPanel` is constructed and cleared when it is destroyed.

---

### Step 3.4 — Verify the event binding in DiscoDebugPanel

Confirm that `DiscoDebugPanel` has the event binding for `EVT_DEBUG_TTS_STATE` in its constructor, as specified in the Debug tab spec Section 9.7:

```cpp
Bind(EVT_DEBUG_TTS_STATE, [this](wxCommandEvent& e) {
    SetTTSActive(e.GetInt() != 0);
});
```

**If this binding is missing:** Add it. Without the binding, the event arrives at the panel but is silently discarded.

---

### Step 3.5 — Add temporary diagnostic instrumentation to SetTTSActive()

Add a `wxLogDebug` call inside `SetTTSActive()` to confirm it is being reached:

```cpp
void DiscoDebugPanel::SetTTSActive(bool active) {
    wxLogDebug("SetTTSActive called: %s", active ? "true" : "false");
    m_ttsLight->SetConnected(active);
    m_ttsStatusLabel->SetLabel(active ? wxT("Speaking") : wxT("Idle"));
    m_ttsStatusLabel->SetForegroundColour(
        active ? wxColour(0, 204, 68) : m_currentTheme.textSecondary
    );
    m_ttsStatusLabel->Refresh();
}
```

Run the application, speak in banter mode, and check debug output.

- **If the log appears with `true`:** `SetTTSActive` is being called. The bug is in the UI update itself. Check that `m_ttsLight->SetConnected()` calls `Refresh()` on the light panel and that the light panel's `OnPaint` is correctly bound.
- **If the log never appears:** The call is never reaching `SetTTSActive`. Recheck Step 3.3.

---

### Step 3.6 — Test Step 3 fix

With DCS running the F-4E mission:

1. Switch to the Debug tab. Select `Educational Mode`.
2. Speak: *"how do I start the engines?"*
3. Received textbox should show the transcription.
4. While TTS audio plays through the speakers, the TTS light should turn **green** and the status text should read `Speaking`.
5. When TTS finishes, the light should return to **red** and the status text should read `Idle`.

Repeat with `Banter Mode` selected and any spoken input.

**Pass criteria:** TTS light transitions green while audio plays, red when silent. The transition is visible in real time.

---

## Post-Fix Verification Checklist

After all three bug tracks are resolved, perform this end-to-end verification with the F-4E mission running in DCS:

| # | Test | Expected Result | Pass? |
|---|---|---|---|
| 1 | Launch Disco, wait 5 seconds | Connection tab: green light, `F-4E` in Aircraft Module field | |
| 2 | Debug tab — select any mode — observe DCS-BIOS Code box | Box is empty and silent (no flooding) | |
| 3 | Debug tab — select `Educational Mode` — speak *"how do I use the radar?"* | Received box shows transcription; TTS light goes green then red; audio heard | |
| 4 | Debug tab — select `Direct Pilot Control` — speak *"master arm on"* | Received box shows transcription; DCS-BIOS Code box shows `UFC_MASTER_ARM 1` (or equivalent); in-game master arm activates | |
| 5 | Debug tab — select `Banter Mode` — speak any phrase | Received box shows transcription; TTS light goes green then red; banter heard in speakers | |
| 6 | View menu — switch to Dark Mode | All panels update: dark background, white text, text boxes dark, DCS-BIOS text blue-accented | |
| 7 | Exit and relaunch | Previously selected theme and mode checkbox states are restored from saved preferences | |

---

## Summary of Root Causes

| Bug | Root Cause | Fix Location |
|---|---|---|
| DCS-BIOS Code box flooding | Inbound DCS-BIOS export frame "dropped" logger incorrectly routed to `AppendDCSBIOS()` | Remove the `AppendDCSBIOS()` / event post call from the frame drop logging path; add it only to the outbound command send path |
| Aircraft Module "None Detected" | Address `0x0000` (AircraftName) not registered with the export parser, or parser sync/string extraction bug, or UI update not on main thread | Register address `0x0000` with the parser; fix string extraction; marshal UI update via `wxQueueEvent` |
| TTS light stays red | `SetTTSActive()` is never called because: TTS is not producing audio (device/config issue), or TTS produces audio but the start/stop signal is not posted to the debug panel | Fix TTS device config; add `wxQueueEvent(EVT_DEBUG_TTS_STATE)` at TTS playback start and end; ensure event binding exists in `DiscoDebugPanel` |

---

*End of Debugging Plan — Disco Flight Assistant v1.0*
