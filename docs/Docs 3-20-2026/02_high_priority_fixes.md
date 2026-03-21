# High Priority Fixes — Disco Flight Assistant
**Priority:** 🟠 High  
**Fixes:** 4, 5  
**Prerequisite:** Complete all fixes in `01_critical_fixes.md` first.

These fixes restore features that are implemented in data files but unreachable due to missing wiring or wrong configuration keys.

---

## Fix 4 — Load `f4e_queries.json` (Telemetry Query Intents)

### Problem
`data/intents/f4e_queries.json` contains 5 `QueryState` intents (fuel, speed, altitude, heading, status). These intents are fully defined but **never loaded** — `IntentPipeline::LoadAircraftIntents()` only maps `"F-4E-45MC"` to `f4e_intents.json`. As a result, asking `"what is my fuel state"` returns `Unknown` even though `InformationMode` has full handlers for all telemetry queries.

### Files to Edit
- `src/conversation/IntentPipeline.cpp`

### Step-by-Step Instructions

**Step 4.1 — Open `IntentPipeline.cpp` and find `LoadAircraftIntents()`**

Locate the method `IntentPipeline::LoadAircraftIntents(const std::string& aircraft)`. It likely contains a map or switch that resolves the aircraft name to a file path, e.g.:

```cpp
static const std::unordered_map<std::string, std::string> kIntentFiles = {
    { "F-4E-45MC", "data/intents/f4e_intents.json" },
    // ...
};
```

And then calls something like `phraseResolver_->Load(filePath)` or `LoadIntentsFromFile(filePath)`.

**Step 4.2 — Identify the load mechanism**

Determine how the existing intent file is loaded. There are two likely patterns:

- **Pattern A:** A single `Load()` call that replaces all entries — you will need a second `LoadAdditional()` or `Merge()` call.
- **Pattern B:** An `Append()` or additive load that merges entries — you can simply call `Load()` again with the second file.

Check `PhraseResolver.h` for the available API (`Load`, `Append`, `Merge`, or similar).

**Step 4.3 — Load the queries file after the intents file**

After the existing intent file load, add a second load for the queries file. The exact implementation depends on the pattern found in Step 4.2.

If `PhraseResolver` has an additive load (e.g. `AppendFromFile` or similar):
```cpp
// Load primary intents
phraseResolver_->Load("data/intents/f4e_intents.json");

// Load query intents — these handle telemetry questions (fuel, speed, altitude, etc.)
phraseResolver_->AppendFromFile("data/intents/f4e_queries.json");
LOG_INFO("IntentPipeline: loaded f4e_queries.json query intents.");
```

If `PhraseResolver` only has a single `Load()` that replaces all entries, **merge the two JSON files** into a helper function instead:
```cpp
// Merge both intent files and load the combined set
auto mergedIntents = MergeIntentFiles(
    "data/intents/f4e_intents.json",
    "data/intents/f4e_queries.json"
);
phraseResolver_->LoadFromVector(mergedIntents);
```

> **Note for Copilot:** Prefer modifying the load call rather than merging the JSON files on disk, to keep data files separate and maintainable.

**Step 4.4 — Verify `QueryState` intents dispatch to `InformationMode`**

Check `IntentPipeline::Dispatch()` (or the equivalent routing switch). Confirm there is a `case IntentType::QueryState:` branch that calls `informationMode_->HandleQuery(intent)` or similar. If it is missing or stubbed, add it:

```cpp
case IntentType::QueryState:
    if (informationMode_) {
        informationMode_->HandleQuery(intent);
    }
    break;
```

**Step 4.5 — Build and verify**

Build the project. Then in a live DCS session, speak a query such as `"what is my altitude"` or `"fuel state"`. The log should show:
- A resolved `QueryState` intent (not `Unknown`).
- `InformationMode` producing a spoken response with the live telemetry value.

---

## Fix 5 — Fix `config.json` DCS Port Keys

### Problem
`data/config/config.json` has these keys under `"dcs"`:
```json
"send_port": 7778,
"receive_port": 5010
```
Both the key names and port numbers are wrong. The C++ code reads:
- `"dcs.export_port"` (defaulting to `7779`) — the port Disco **receives** DCS telemetry on
- `"dcs.command_port"` (defaulting to `7780`) — the port Disco **sends** clicks to

Because neither key exists in config.json, the application always silently falls back to the hardcoded defaults. This is currently harmless (the defaults are correct), but it means:
- The config file is misleading and will confuse anyone troubleshooting port issues.
- If defaults are ever changed in code without updating the config, the mismatch will be silent.

### Files to Edit
- `data/config/config.json`

### Step-by-Step Instructions

**Step 5.1 — Open `data/config/config.json`**

Locate the `"dcs"` object. It currently looks similar to:
```json
"dcs": {
    "host": "127.0.0.1",
    "send_port": 7778,
    "receive_port": 5010,
    ...
}
```

**Step 5.2 — Replace the wrong port keys with the correct ones**

Remove `"send_port"` and `"receive_port"` and add the correct keys:
```json
"dcs": {
    "host": "127.0.0.1",
    "export_port": 7779,
    "command_port": 7780
}
```

| Old key | Old value | New key | New value | Meaning |
|---------|-----------|---------|-----------|---------|
| `send_port` | 7778 | `export_port` | 7779 | UDP port Disco listens on for DCS telemetry |
| `receive_port` | 5010 | `command_port` | 7780 | UDP port Disco sends click commands to DCS |

> **Why these names?** `"dcs.export_port"` matches the key name the C++ code reads (`config_->Get<int>("dcs.export_port", 7779)`). Using the same name eliminates the fallback dependency.

**Step 5.3 — Check for any other stale keys in config.json**

While in config.json, check the `"asr"` section. It may contain:
```json
"asr": {
    "engine": "whisper",
    ...
}
```
The actual ASR engine is Sherpa-ONNX, not Whisper. Update or add a comment:
```json
"asr": {
    "engine": "sherpa-onnx",
    ...
}
```
> **Note:** This is cosmetic — the `engine` key is not read by production code — but it prevents future confusion during troubleshooting.

**Step 5.4 — Validate JSON syntax**

After editing, validate the JSON file syntax using any JSON linter or by running:
```bash
python -m json.tool data/config/config.json
```
Fix any syntax errors before building.

**Step 5.5 — Build and verify**

Build and launch Disco. Check `logs/disco.log` for DCS port initialization lines. Confirm the ports logged match `7779` (receive) and `7780` (send). There should be no `"falling back to default"` style warnings.

---

## Post-High-Priority Verification

After completing Fixes 4 and 5:

- [ ] Speaking `"what is my fuel state"` or `"altitude"` produces a spoken telemetry response.
- [ ] `logs/disco.log` shows both `f4e_intents.json` and `f4e_queries.json` loaded.
- [ ] `data/config/config.json` validates as well-formed JSON.
- [ ] Port values in the Disco connection panel (Connection tab) show `7779` / `7780`.
- [ ] No regression in direct control commands (e.g. `"gear up"` still works).
