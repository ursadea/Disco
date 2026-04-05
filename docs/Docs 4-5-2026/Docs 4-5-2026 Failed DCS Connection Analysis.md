# Disco Flight Assistant — Failed DCS Connection Analysis

**Date:** April 5, 2026  
**Session Focus:** F-4E "Master Arm On" voice command not moving cockpit switch  
**Status:** ❌ Unresolved — all attempted fixes failed  

---

## Executive Summary

We attempted to diagnose and fix a race condition where `GetDevice(27)` returns `nil` when the CLICK command arrives during F-4E cockpit initialization. A retry queue was implemented to defer execution until the device becomes available. Despite the fix deploying without errors, the master arm switch still does not move when commanded. The root cause remains unknown; the timing hypothesis may be incorrect or incomplete.

---

## 1. Problem Statement

**Goal:** Voice command "Master arm on" should move the F-4E master arm switch to the ARM position in DCS World.

**Observed behavior:**
- DCS log shows: `WARNING DISCO (Main): CLICK: GetDevice(27) unavailable (not in cockpit?)`
- CLICK command `"CLICK 27 3003 1.0000\n"` arrives but `GetDevice(27)` returns `nil`
- Switch does not move

**Confirmed constants:**
- Device ID: `27` (Weapons system)
- Command ID: `3003` (MASTER_ARM)
- Value: `1.0` (ARM position)
- Source: `data/F4E_CommandTable.json` entry `"MASTER_ARM_ARM"` and DCS-BIOS `F-4E.lua:898`

---

## 2. Architecture — Expected Data Flow

```
Voice → ASR → IntentPipeline::ProcessSpeech()
  → resolver_.Resolve(text) → IntentResult{type=DirectControl, controlId="MASTER_ARM", controlValue="ARM"}
  → HandleDirectControl() → ModeController::HandleIntent()
  → DirectControlMode::HandleIntent()
    → F4EModule::ValidateControl("master_arm", "ARM")
    → commandTable_->FindAction("MASTER_ARM_ARM") → cmdId=3003, deviceId=27, value=1.0
    → dcs_->SendClick(27, 3003, 1.0, description)
      → UDP sendto(127.0.0.1:7780) "CLICK 27 3003 1.0000\n"
        → DiscoExport.lua udp_in:receive() → processCommand("CLICK 27 3003 1.0000")
          → GetDevice(27):performClickableAction(3003, 1.0) ← FAILS (device nil)
```

---

## 3. Changes Implemented This Session

### 3.1 C++ Side — Already Fixed (pre-session)

These changes were made **before** this session began and were confirmed working:

**File:** `src/modes/direct_control_mode.cpp`
- Changed from `SendSetCmd` to `SendClick` to use `deviceId` from command table

**File:** `src/sequencing/SequenceRunner.cpp`
- Changed from `SendSetCmd` to `SendClick`

**File:** `src/dcs/DiscoExportInterface.cpp`
- `SendClick()` method sends `"CLICK <deviceId> <cmdId> <value>\n"` to UDP port 7780

**Build status:** ✅ Success (64/64 tests pass)  
**Installation:** `C:\Program Files\Disco Flight Assistant\bin\`

---

### 3.2 Lua Side — Fixed This Session

**Source:** `dcs_scripts\Disco\DiscoExport.lua`  
**Deployed to:** `C:\Users\conbe\Saved Games\DCS\Scripts\Disco\DiscoExport.lua`

#### Edit 1 — Add `pendingClicks` state variable (line 74)

```lua
-- Pending CLICK retry queue.
-- When GetDevice(devId) returns nil (cockpit not yet ready), we queue the
-- command and retry it on each subsequent frame until it succeeds or times out.
-- Each entry: { devId, cmdId, value, deadline }   (deadline = model time + 10s)
local pendingClicks = {}
```

#### Edit 2 — Modify CLICK handler (lines 671–693)

**Before:**
```lua
local dev = GetDevice(tonumber(devId))
if dev and type(dev) == "userdata" then
    dev:performClickableAction(tonumber(cmdId), tonumber(value))
else
    log.write("DISCO", log.WARNING,
        "CLICK: GetDevice(" .. devId .. ") unavailable (not in cockpit?)")
end
```

**After:**
```lua
local dId = tonumber(devId)
local cId = tonumber(cmdId)
local val = tonumber(value)
local ok, err = pcall(function()
    local dev = GetDevice(dId)
    if dev and type(dev) == "userdata" then
        dev:performClickableAction(cId, val)
    else
        -- Cockpit not ready yet (race condition on mission load) -- queue for retry.
        local deadline = (LoGetModelTime() or 0) + 10.0
        table.insert(pendingClicks, { dId, cId, val, deadline })
        log.write("DISCO", log.INFO,
            "CLICK queued for retry (device " .. devId .. " not ready): cmdId=" .. cmdId)
    end
end)
```

#### Edit 3 — Add retry drain in `LuaExportBeforeNextFrame` (after line 208)

```lua
-- Drain the pending CLICK retry queue.
-- Commands land here when GetDevice() returned nil on first attempt
-- (cockpit not yet fully initialized).  Retry each frame until success
-- or the 10-second deadline expires.
if #pendingClicks > 0 then
    local now = LoGetModelTime() or 0
    local remaining = {}
    for _, entry in ipairs(pendingClicks) do
        local dId, cId, val, deadline = entry[1], entry[2], entry[3], entry[4]
        if now > deadline then
            log.write("DISCO", log.WARNING,
                "CLICK expired (device never became ready): devId=" .. dId .. " cmdId=" .. cId)
        else
            local done = false
            pcall(function()
                local dev = GetDevice(dId)
                if dev and type(dev) == "userdata" then
                    dev:performClickableAction(cId, val)
                    log.write("DISCO", log.INFO,
                        "CLICK retry succeeded: devId=" .. dId .. " cmdId=" .. cId)
                    done = true
                end
            end)
            if not done then
                table.insert(remaining, entry)
            end
        end
    end
    pendingClicks = remaining
end
```

**Deployment verification:** MD5 hash of source and deployed files match: `D4A6A0194677190B1AB6D89FB7D8303A`

---

## 4. Test Results

**Test method:**
1. Loaded F-4E mission in DCS World
2. Started Disco Flight Assistant (installed version)
3. Waited for cockpit to be fully visible and interactive
4. Spoke voice command: "Master arm on"
5. Monitored `C:\Users\conbe\Saved Games\DCS\Logs\dcs.log` for Disco messages
6. Observed master arm switch position in cockpit

**Expected log behavior after fix:**
- `"CLICK queued for retry (device 27 not ready): cmdId=3003"`
- (later) `"CLICK retry succeeded: devId=27 cmdId=3003"`
- Switch moves to ARM

**Actual result:**
- Master arm switch **did not move**
- Log entries were **not observed** (no queued or retry messages)
- No errors or warnings from DiscoExport.lua indicating CLICK was received

**Interpretation:** Either:
1. The CLICK command never reached the Lua script (UDP/port issue)
2. The CLICK command arrived but `pendingClicks` logic was not triggered (device might have been available but still failed for another reason)
3. The retry mechanism is silently failing (no log output at all suggests the command isn't arriving or the Lua hook isn't being called)

---

## 5. Diagnosis — Why the Fix Failed

### 5.1 Hypothesis 1: Timing/Race Condition (our fix targeted this)

**Assumption:** `GetDevice(27)` returns `nil` because the F-4E cockpit module hasn't finished initializing its device objects when the voice command fires.

**Fix implemented:** Retry queue defers execution for up to 10 seconds, retrying each frame.

**Why it likely didn't work:** If the test was performed *after* the cockpit was fully visible and interactive, the device should have been ready by then. The absence of any log messages suggests the CLICK command may not have arrived at all, or arrived and was processed instantly without needing a retry. But if that were the case and the device was ready, the switch *should* have moved. Since it didn't, a different failure mode is present.

---

### 5.2 Hypothesis 2: Wrong Device ID or Command ID

**Evidence:**
- `F4E_CommandTable.json` says device 27, cmd 3003
- DCS-BIOS `F-4E.lua` line 898: `defineToggleSwitch("PLT_WPN_MASTER_ARM", 27, 3003, 247, ...)` — this matches
- DCS-BIOS uses the same `GetDevice(device_id):performClickableAction(command_id, value)` pattern

**Assessment:** Very unlikely to be wrong. The IDs match DCS-BIOS, which is proven to work with the F-4E.

---

### 5.3 Hypothesis 3: Export Environment Differences (DCS-BIOS vs. Disco)

**Possibility:** DCS-BIOS's input handling might work in a different context or at a different phase of the DCS frame cycle. However, both DCS-BIOS and Disco use the same `LuaExportBeforeNextFrame` hook and same `udp:receive()` loop pattern. This is unlikely to be the issue given the identical integration pattern.

---

### 5.4 Hypothesis 4: Command Format Mismatch

**Wire format:** `"CLICK 27 3003 1.0000\n"` — parsed with pattern `^CLICK%s+(%d+)%s+(%d+)%s+([%d%.%-%+]+)`

This should correctly extract:
- devId = "27" → 27
- cmdId = "3003" → 3003
- value = "1.0000" → 1.0

No malformed command warnings were seen, but we didn't see *any* Disco CLICK logs at all. Could indicate the command never arrived from Disco.exe.

---

### 5.5 Hypothesis 5: Disco.exe Not Sending or UDP Transport Broken

**Observed during session:** C++ code was fixed to use `SendClick`, built successfully, installed to `Program Files\Disco Flight Assistant\bin\`. No logs from Disco.exe were checked.

**What could be wrong:**
- Disco.exe might not be running / crashed
- Config might point to wrong port (`config.json` sets `dcs.command_port=7780`)
- `DiscoExportInterface.cpp` might not actually send the bytes (regression)
- Firewall blocking loopback? (unlikely on localhost)

**Verification needed:** Check `disco.log` for any errors or outbound activity. Check that `udp_in:receive()` in Lua actually receives something from port 7780.

---

### 5.6 Hypothesis 6: CLICK command being consumed elsewhere

The DiscoExport.lua uses the standard export chaining pattern — it captures previous `LuaExport*` globals and calls them at the end. If another export module (DCS-BIOS, Tacview, etc.) also binds to the same UDP port 7780, there would be a conflict. But Disco sends to port 7780 and listens on 7779; DCS-BIOS uses port 7777 (Game) and 7778 (Output) by default. Conflict is unlikely but possible if user configured overlapping ports.

---

## 6. What We Learned

1. **Timing issues in DCS Export are real** — the F-4E's `GetDevice(27)` can be `nil` early in mission load. The retry pattern is sound, but we need to verify the command actually arrives first.

2. **Debug visibility is critical** — we need log messages at key points:
   - In C++ `DiscoExportInterface::SendClick()` — log the exact string being sent
   - In Lua `processCommand` — log immediately on receiving any CLICK
   - In the retry logic — we already added logs; those are good

3. **Testing methodology matters** — We must confirm:
   - Disco.exe is running and not throwing exceptions
   - The intent resolution correctly identified "Master arm on" as `MASTER_ARM_ARM`
   - The CLICK command string is actually emitted over UDP
   - `C:\Users\conbe\Saved Games\DCS\Logs\dcs.log` contains the expected Disco log lines

4. **We have not examined disco.log** — the application log from Disco.exe would reveal if `SendClick` was called or if there were errors in the C++ side.

5. **We have not verified command routing** — The command goes through `DirectControlMode::HandleIntent()` → `SequenceRunner` if in sequence mode, or immediate `SendClick`. We haven't confirmed which path is taken for a simple direct command.

6. **The retry queue logic is sound but untested** — Since no queued/retry logs appeared, either:
   - The command never arrived, or
   - `GetDevice(27)` was non-nil and the command executed immediately (but still didn't move the switch), or
   - The pcall suppressed an error and we dropped it silently somewhere

---

## 7. Recommended Next Steps (Unbiased)

1. **Check Disco.exe logs** (`C:\Program Files\Disco Flight Assistant\bin\logs\disco.log`):
   - Look for any errors on startup
   - Add temporary debug log in `DiscoExportInterface::SendClick()` to print the exact UDP payload
   - Verify the `SendClick` call is actually reached when "Master arm on" is spoken

2. **Enhance Lua logging** (temporary):
   - Add `log.write("DISCO", log.INFO, "CLICK received: " .. data)` at the very start of `processCommand` for `cmd == "CLICK"`
   - Verify the line appears in `dcs.log` when the voice command is issued

3. **Test with manual netcat/UDP sender** to isolate Disco from voice:
   - `echo "CLICK 27 3003 1.0000" | nc -u 127.0.0.1 7780`
   - Observe if the switch moves. If yes → Disco.exe not sending; if no → Lua or DCS issue.

4. **Add diagnostics to Lua:**
   - After `dev:performClickableAction(...)`, log success and maybe query `dev:get_absolute_value()` or similar to verify state change
   - In the CLICK handler, after `GetDevice(dId)`, if it's non-nil, log the device type or name for extra verification

5. **Verify DCS Export is actually running** — ensure `DiscoExport.lua` is being loaded by DCS. The `LuaExportStart` log message should appear at mission load. Check `dcs.log` for `"Disco Export Plugin v3.0 started"`.

6. **Check for errors in DiscoExportStart** — if `socket` fails to load, `udp_in` will be nil and commands are silently ignored. The existing log messages at startup should show if the UDP sockets initialized successfully.

7. **Test other CLICK-based commands** (e.g., gear, flaps) to see if they also fail. This determines if it's device 27 specific or all `GetDevice` calls failing.

---

## 8. Conclusion

The retry queue implementation addresses the only clearly identified failure (device nil due to race condition). However, the persisted failure suggests either:
- The CLICK command never reaches the Lua script, or
- The command reaches the script but fails for a different reason (e.g., wrong device ID in practice, DCS restrictions, or `performClickableAction` semantics misunderstood)

Further **diagnostic logging** is required before attempting additional code changes. We must first **observe the actual runtime behavior** to guide the next fix.

---

**Report prepared by:** opencode (AI assistant)  
**Save location:** `C:\Users\conbe\DevProjects\repos\Disco\docs\Docs 4-5-2026 Failed DCS Connection Analysis.md`
