# Checklist Mode — Implementation Plan (Format A Only)

**Feature:** Mode 7 — Interactive Checklists  
**Status:** UI checkbox added (build passes). Behaviour wiring in progress.  
**Primary data source:** `data/checklists/F-4E_CheckLists.json` (now normalized to Format A)  
**Checklist schema:** `ChecklistDefinition::LoadFromFile()` in `src/sequencing/ChecklistDefinition.cpp`

---

## 1) Single supported checklist JSON format

Disco will support **one checklist file schema only** (Format A):

```json
{
  "id": "f4e_engine_start",
  "name": "Engine Start Checklist",
  "aircraft": "F-4E-45MC",
  "preamble": "Engine start checklist. Acknowledge each item.",
  "items": [
    { "id": "item_battery", "challenge": "Battery", "response": "ON" }
  ]
}
```

### Rules
- No alternate or legacy parser path.
- No top-level `"checklists"` object support.
- Every checklist file in `data/checklists/` must match this schema.

---

## 2) Naming + trigger mapping strategy

Checklist trigger phrases resolve to a `resource_id`, which maps to checklist file IDs.

| Checklist ID (`resource_id`) | Suggested file | Voice trigger phrases |
|---|---|---|
| `f4e_master_checklist` | `F-4E_CheckLists.json` | "f4e checklist", "master checklist", "run f4e checklist" |
| `f4e_engine_start` | `f4e_engine_start.json` | "engine start checklist", "start checklist" |
| `landing_checklist_f4e` | `landing_checklist_f4e.json` | "landing checklist", "run landing checklist" |

> Additional checklists should be added as separate Format-A files with unique IDs.

---

## 3) Step-by-step implementation

### Step 1 — Keep `ChecklistDefinition` strict (Format A only)

**Files:**
- `src/sequencing/ChecklistDefinition.h`
- `src/sequencing/ChecklistDefinition.cpp`

No new format loader is needed. Keep:
```cpp
static bool LoadFromFile(const std::string& path, ChecklistDefinition& out);
```

Validation to enforce:
- Required keys: `id`, `name`, `items`
- `items` must be array of objects with `challenge` + `response` keys
- Optional keys: `aircraft`, `preamble`

---

### Step 2 — Add `ChecklistLibrary` that loads only Format A files

**New files:**
- `src/sequencing/ChecklistLibrary.h`
- `src/sequencing/ChecklistLibrary.cpp`

```cpp
class ChecklistLibrary {
public:
    bool LoadDirectory(const std::string& dir); // scans *.json, uses LoadFromFile only
    const ChecklistDefinition* Find(const std::string& id) const;
    std::vector<std::string> GetIds() const;

private:
    std::unordered_map<std::string, ChecklistDefinition> library_;
};
```

Behavior:
- Scan `data/checklists/*.json`
- For each file: call `ChecklistDefinition::LoadFromFile`
- If file is invalid, log warning and continue

---

### Step 3 — Wire checklist intents to IDs

**File:** `data/intents/f4e_intents.json`

Add `StartChecklist` entries that map to real loaded checklist IDs.

Example:
```json
{
  "name": "f4e_master_checklist",
  "type": "StartChecklist",
  "resource_id": "f4e_master_checklist",
  "phrases": [
    "f4e checklist",
    "master checklist",
    "run f4e checklist"
  ],
  "response": null
}
```

---

### Step 4 — Wire `ChecklistLibrary` into `Application`

**Files:**
- `src/core/application.h`
- `src/core/application.cpp`

In `InitializeSequencing()`:
1. Create `checklistLibrary_`
2. Load `data/checklists`
3. Create `ChecklistManager`
4. Create `IntentPipeline` with `ChecklistLibrary*`

---

### Step 5 — Update `IntentPipeline::HandleStartChecklist()`

**Files:**
- `src/conversation/IntentPipeline.h`
- `src/conversation/IntentPipeline.cpp`

Use library lookup instead of per-call file path guessing:

```cpp
const ChecklistDefinition* def = library_ ? library_->Find(result.resourceId) : nullptr;
if (!def) { Speak("I don't have that checklist."); return; }
if (!checklist_->Start(*def)) { Speak("A checklist is already running."); }
```

---

### Step 6 — Keep narrative handling in `ChecklistManager`

If an item has `response == ""`, treat as informational/narrative:
- Speak challenge text
- Auto-advance after short delay
- No pilot acknowledgement required

(Implementation in `ChecklistManager::ReadCurrentItem()` / `AdvanceOrComplete()`.)

---

### Step 7 — Checklist mode gate from UI checkbox

**Files:**
- `src/ui/DiscoModePanel.h`
- `src/conversation/IntentPipeline.h/.cpp`
- `src/core/application.cpp`

- Expose `DiscoModePanel::IsChecklistEnabled()`
- Add `IntentPipeline::SetChecklistEnabled(bool)`
- In dispatch:
  - if disabled: speak "Checklists are disabled. Enable them in the Mode tab."
  - if enabled: run normal checklist start path

---

### Step 8 — Ensure checklist UI panel is active

**Files:**
- `src/ui/MainFrame.cpp`
- `src/ui/ChecklistPanel.h/.cpp`

Instantiate and add `ChecklistPanel` tab so `CHECKLIST_UPDATE` events are visible.

---

### Step 9 — Add `AbortChecklist` intent path

**Files:**
- `src/conversation/IntentResult.h`
- `src/conversation/IntentPipeline.cpp`
- `data/intents/f4e_intents.json`

Add voice triggers:
- "abort checklist"
- "stop checklist"
- "cancel checklist"

Dispatch to `checklist_->Abort()`.

---

## 4) Data flow (Format A only)

```
Pilot says: "Run f4e checklist"
    -> ASR transcript
    -> IntentPipeline Resolve() => StartChecklist, resource_id=f4e_master_checklist
    -> ChecklistLibrary::Find("f4e_master_checklist")
    -> ChecklistManager::Start(def)
    -> UIEventQueue CHECKLIST_UPDATE
    -> ChecklistPanel renders progress
```

---

## 5) Files to modify/create

| File | Action |
|---|---|
| `src/ui/DiscoModePanel.h` | ✅ Done (`m_chkChecklist`) + add `IsChecklistEnabled()` |
| `src/ui/DiscoModePanel.cpp` | ✅ Done (row + prefs) |
| `data/checklists/F-4E_CheckLists.json` | ✅ Converted to Format A |
| `src/sequencing/ChecklistLibrary.h/.cpp` | CREATE |
| `src/core/application.h/.cpp` | MODIFY (library lifecycle + wiring) |
| `src/conversation/IntentPipeline.h/.cpp` | MODIFY (library pointer + enable gate + abort intent) |
| `data/intents/f4e_intents.json` | MODIFY (StartChecklist + AbortChecklist intents) |
| `src/ui/MainFrame.cpp` | MODIFY (instantiate `ChecklistPanel`) |
| `src/ui/ChecklistPanel.h/.cpp` | VERIFY/ADJUST rendering if needed |
| `CMakeLists.txt` | MODIFY (new source files) |

---

## 6) Testing

Add GTests:

1. `test_checklist_definition.cpp`
   - Valid Format-A parse
   - Missing required keys fail
   - Empty `response` narrative items parse

2. `test_checklist_library.cpp`
   - Loads multiple Format-A files
   - `Find(id)` success/failure

3. `test_checklist_manager.cpp`
   - Start/advance/complete transitions
   - Narrative auto-advance
   - Abort behavior

---

## 7) Priority order

1. Convert all checklist data to Format A (done for `F-4E_CheckLists.json`)  
2. Add `ChecklistLibrary` (Format A load only)  
3. Wire library into `Application` and `IntentPipeline`  
4. Add checklist intents in `f4e_intents.json`  
5. Add checklist enable/disable gate  
6. Ensure `ChecklistPanel` is visible and fed by `CHECKLIST_UPDATE`  
7. Add unit tests
