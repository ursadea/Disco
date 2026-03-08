# src/sequencing - Sequences and Checklists (NEW)

## This is ACTIVE - Do NOT use src/sequences (legacy)

## Key Files
- `SequenceDefinition/Runner.h/cpp` - Sequence execution
- `ChecklistDefinition/Library/Manager.h/cpp` - Checklist system

## Data Formats

**Checklist (REQUIRED):**
```json
{"id": "f4e_cold_start", "name": "...", "items": [{"challenge": "Battery", "response": "ON"}]}
```

**Sequence:**
```json
{"id": "...", "steps": [{"action": "LANDING_GEAR_TOGGLE", "delay_ms": 500}]}
```

## Essential Patterns

**Load & Run Checklist:**
```cpp
ChecklistLibrary library;
library.LoadFromDirectory("data/checklists/");
auto checklist = library.GetChecklist("f4e_cold_start");
ChecklistManager manager;
manager.StartChecklist(checklist);
manager.AcknowledgeCurrentItem();  // User progression
```

**Run Sequence:**
```cpp
SequenceRunner runner(exportInterface_);
runner.RunSequence(sequence);  // Sends DCS commands with delays
```

**UI Integration:**
```cpp
// ChecklistManager emits events
auto state = manager.GetUIState();  // {checklist, currentIndex, isComplete}
eventQueue_->push(EventType::ChecklistStateChanged, state);
```

## Common Errors
❌ `#include "sequences/sequence_runner.h"` (legacy)
❌ Old format: `{"checklist": "...", "steps": [...]}`
✅ `#include "sequencing/SequenceRunner.h"`
✅ Modern format: `{"id": "...", "items": [{"challenge": "...", "response": "..."}]}`

## Current Gaps
- Sequence execution to DCS needs completion
- Not all sequences in modern format
- Legacy src/sequences still exists (ignore it)

## When Adding Code
1. Use ChecklistDefinition format: `id`, `name`, `items[]`
2. Ensure SequenceRunner has DiscoExportInterface
3. Never reference src/sequences/
4. Validate JSON schemas
5. Emit UI events for state changes
