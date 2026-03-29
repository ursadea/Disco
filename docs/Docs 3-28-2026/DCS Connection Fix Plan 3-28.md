# DCS Connection Bug Fix Plan

## Executive Summary

The "No connection to DCS" bug is caused by a **port configuration mismatch** and **dead code confusion**. The application attempts to connect using legacy DCS-BIOS ports (5010/7778) while the Lua plugin listens on custom JSON export ports (7779/7780).

---

## Bug Analysis

### Root Causes Identified

| Issue | Severity | Description |
|-------|----------|-------------|
| **Port Configuration Mismatch** | 🔴 Critical | `DCSManager` reads wrong config keys (`send_port`/`receive_port`) instead of correct keys (`export_port`/`command_port`) |
| **Dead Code Path Active** | 🟠 High | `DCSManager` + `DCSConnection` (DCS-BIOS pathway) exists but is never used; actual integration uses `DiscoExportInterface` |
| **Placeholder Argument Numbers** | 🟡 Medium | All argument numbers in `DiscoArguments.lua` are `???` placeholders, blocking RWR awareness feature |

### Architecture Diagram

```mermaid
graph LR
    subgraph "Current State - BROKEN"
        DCS[DCS World] -->|JSON UDP 7779| ExportIF[DiscoExportInterface]
        Disco[Disco.exe] -.->|Tries UDP 5010/7778| DeadCode[DCSManager ❌]
    end
    
    subgraph "Intended State - FIXED"
        DCS2[DCS World] -->|JSON UDP 7779| ExportIF2[DiscoExportInterface ✅]
        Disco2[Disco.exe] -->|CLICK cmds UDP 7780| DCS2
    end
```

---

## Fix Plan

### Phase 1: Critical Bug Fixes (Priority)

#### Task 1.1: Fix Port Configuration in DCSManager
**File:** `src/dcs/dcs_manager.cpp`:

```cpp
// CURRENT (BROKEN):
int send_port = config_.Get<int>("dcs.send_port", 7778);
int receive_port = config_.Get<int>("dcs.receive_port", 5010);

// FIXED:
int send_port = config_.Get<int>("dcs.command_port", 7780);    // Disco → DCS
int receive_port = config_.Get<int>("dcs.export_port", 7779);   // DCS → Disco
```

**Verification:** Check logs show correct port binding after fix.

---

#### Task 1.2: Remove or Deprecate Dead Code
**Files:** `src/dcs/dcs_manager.h`, `src/dcs/dcs_manager.cpp`, `src/dcs/control_definitions.*`

**Options:**
- **Option A (Recommended):** Mark as deprecated, document that `DiscoExportInterface` is the active pathway
- **Option B (Aggressive):** Remove dead code entirely after confirming no dependencies

**Rationale:** Dead code causes confusion and maintenance burden. The custom JSON export interface (`DiscoExportInterface`) is production-ready.

---

### Phase 2: Feature Completion

#### Task 2.1: Discover Real Argument Numbers for DiscoArguments.lua

**Procedure:**

1. **Install Witchcraft mod** in DCS (or use built-in Lua console)
2. **Load F-4E mission** with RWR powered on
3. **Run discovery script** from Disco:
   ```lua
   -- Send DEBUG_DUMP command to port 7780
   for i=0,999 do
     local v = GetDevice(0):get_argument_value(i)
     if v and math.abs(v) > 0.001 then
       log.write("DISCO_ARG", log.INFO, "arg["..i.."] = "..string.format("%.4f",v))
     end
   end
   ```
4. **Trigger cockpit changes** (flip switches, press buttons)
5. **Compare DEBUG_DUMP outputs** to identify changed arguments
6. **Update `DiscoArguments.lua`** with real argument numbers

**Target Arguments to Discover:**
- RWR indicator lights (launch, activity, handoff, unknown, power)
- Master Arm switch
- Landing gear handle
- Flap handle
- Speed brake position
- Radar mode indicators

---

#### Task 2.2: Implement DiscoExportInterface Properly

**Current State:** `DiscoExportInterface` exists but may have incomplete implementation.

**Verification Checklist:**
- [ ] JSON parsing handles nested structure correctly
- [ ] CLICK command sending works (verified via DCS logs)
- [ ] Argument delta detection functions properly
- [ ] Aircraft type auto-detection works
- [ ] Error handling and reconnection logic present

---

### Phase 3: Installer Fixes

#### Task 3.1: Fix Uninstaller Cleanup
**Files:** `DiscoInstaller/uninstaller/engine/UninstallEngine.cpp`

**Required Changes:**
1. Add registry key cleanup:
   - `HKEY_CURRENT_USER\Software\DiscoFlightAssistant`
   - Installation path registry entry
2. Add firewall rule removal:
   ```cpp
   // Remove both inbound and outbound rules
   FirewallManager::RemoveRule(L"DiscoFlightAssistant Inbound");
   FirewallManager::RemoveRule(L"DiscoFlightAssistant Outbound");
   ```

---

## Testing Plan

### Unit Tests
- [ ] Port configuration parsing test
- [ ] JSON telemetry parsing test
- [ ] CLICK command serialization test

### Integration Tests
- [ ] DCS connection establishment (verify UDP handshake)
- [ ] Telemetry reception (verify JSON fields populated)
- [ ] Command execution (verify cockpit response)

### Manual Testing
1. Launch DCS with F-4E mission
2. Start Disco Flight Assistant
3. Verify "Connected to DCS" status in UI
4. Issue voice command: "Master Arm On"
5. Verify switch state changes in cockpit
6. Check `dcs.log` for Disco plugin messages

---

## Success Criteria

| Metric | Target |
|--------|-------|
| DCS Connection Status | Shows "Connected" on startup |
| Voice Command Latency | < 400ms end-to-end |
| Telemetry Update Rate | 20 Hz (50ms intervals) |
| Argument Discovery | All F-4E cockpit args mapped |

---

## Notes for AI Agent

1. **Do NOT modify `DiscoExport.lua`** - It is production-ready and well-tested
2. **Focus on C++ side fixes first** - Lua plugin is not the problem
3. **Argument discovery requires actual DCS installation** - Cannot be automated
4. **Consider backward compatibility** - Some users may have custom configs referencing old keys

---

*Generated: 2026-03-29*
*Version: 1.0*
